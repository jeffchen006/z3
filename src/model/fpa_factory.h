/*++
Copyright (c) 2011 Microsoft Corporation

Module Name:

    fpa_factory.h

Abstract:

    Floating-Point Theory Plugin

Author:

    Christoph (cwinter) 2014-04-23

--*/
#pragma once

#include "ast/seq_decl_plugin.h"
#include "model/model_core.h"
#include "model/value_factory.h"

class fpa_value_factory : public value_factory {
    fpa_util          m_util;
    obj_map<sort, obj_hashtable<expr>*> m_used;
    obj_map<sort, unsigned>             m_next;
    expr_ref_vector                     m_pinned;

    obj_hashtable<expr> & used(sort * s) {
        obj_hashtable<expr> * t = nullptr;
        if (!m_used.find(s, t)) {
            t = alloc(obj_hashtable<expr>);
            m_used.insert(s, t);
        }
        return *t;
    }
    
    virtual app * mk_value_core(mpf const & val, sort * s) {
        SASSERT(m_util.get_ebits(s) == val.get_ebits());
        SASSERT(m_util.get_sbits(s) == val.get_sbits());
        return m_util.mk_value(val);
    }
    
 public:
    fpa_value_factory(ast_manager & m, family_id fid) :
        value_factory(m, fid),
        m_util(m), m_pinned(m) {}

    ~fpa_value_factory() override {
        for (auto & kv : m_used)
            dealloc(kv.m_value);
    }
    
    expr * get_some_value(sort * s) override {
        expr * r;
        if (m_util.is_rm(s))
            r = m_util.mk_round_toward_zero();
        else {
            mpf_manager & mpfm = m_util.fm();
            scoped_mpf q(mpfm);
            mpfm.set(q, m_util.get_ebits(s), m_util.get_sbits(s), 0);
            r = m_util.mk_value(q);
        }
        register_value(r);
        return r;
    }

    bool get_some_values(sort * s, expr_ref & v1, expr_ref & v2) override {
        mpf_manager & mpfm = m_util.fm();

        if (m_util.is_rm(s)) {
            v1 = m_util.mk_round_toward_zero();
            v2 = m_util.mk_round_nearest_ties_to_even();
        }
        else {
            scoped_mpf q(mpfm);
            mpfm.set(q, m_util.get_ebits(s), m_util.get_sbits(s), 0);
            v1 = m_util.mk_value(q);
            mpfm.set(q, m_util.get_ebits(s), m_util.get_sbits(s), 1);
            v2 = m_util.mk_value(q);
        }
        register_value(v1);
        register_value(v2);
        return true;
    }

    expr * get_fresh_value(sort * s) override {
        obj_hashtable<expr> & u = used(s);
        unsigned & n = m_next.insert_if_not_there(s, 0);
        if (m_util.is_rm(s)) {
            while (n < 5) {
                expr * r = nullptr;
                switch (n++) {
                case 0: r = m_util.mk_round_toward_zero(); break;
                case 1: r = m_util.mk_round_nearest_ties_to_even(); break;
                case 2: r = m_util.mk_round_nearest_ties_to_away(); break;
                case 3: r = m_util.mk_round_toward_positive(); break;
                default: r = m_util.mk_round_toward_negative(); break;
                }
                if (!u.contains(r)) {
                    register_value(r);
                    return r;
                }
            }
            return nullptr;
        }
        mpf_manager & mpfm = m_util.fm();
        unsigned limit = m_util.get_sbits(s) >= 32 ? UINT_MAX : (1u << (m_util.get_sbits(s) - 1));
        while (n < limit) {
            scoped_mpf q(mpfm);
            mpfm.set(q, m_util.get_ebits(s), m_util.get_sbits(s), (int)n);
            ++n;
            expr * r = m_util.mk_value(q);
            if (!u.contains(r)) {
                register_value(r);
                return r;
            }
        }
        return nullptr;
    }

    void register_value(expr * e) override {
        sort * s = e->get_sort();
        if (m_util.is_rm(s) || m_util.is_float(s)) {
            m_pinned.push_back(e);
            used(s).insert(e);
        }
    }
    
    app * mk_value(mpf const & x) {
        return m_util.mk_value(x);
    }
};


